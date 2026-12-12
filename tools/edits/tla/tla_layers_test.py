# for: task TLA
"""Envelope layers stress test (12 Dec 2026): after every operation the lane rules must hold (docs/envelope-layers.md).
Usage: python3 tla_layers_test.py <repo>   (needs playwright and /usr/bin/google-chrome)"""
import subprocess,time,sys,os,shutil,json
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/tlat/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8798'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8798','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
JS=r"""(async()=>{const R={},fail=[],sl=ms=>new Promise(r=>setTimeout(r,ms));
 const A=mkTrack('inst','venom','A','#7ad'),B=mkTrack('inst','venom','B','#da7');S.tracks.push(A,B);A.lanes=['vol','pan'];B.lanes=['vol'];
 const clip=(id,start,len,env)=>({id,kind:'midi',start,len,off:0,notes:[],name:id,env:env||{}}),ramp=(n,L,v0,v1)=>Array.from({length:n},(_,i)=>({b:L*i/(n-1),v:v0+(v1-v0)*i/(n-1)}));
 const all=()=>S.tracks.flatMap(t=>(t.clips||[]).map(c=>[t,c]));
 /* the rules */
 const chk=(tag)=>{const bad=m=>fail.push(tag+': '+m),ids=new Set();
  for(const t of S.tracks){const ks=new Set();for(const c of t.clips||[]){for(const k in c.env||{})ks.add(k);for(const k in c.envL||{})ks.add(k);if(c.envCov||c.envFull)bad('old record left on '+c.id)}
   for(const k of ks){if(k.startsWith('p:'))continue;const P=tlLaneP(t,k);for(let i=1;i<P.length;i++)if(P[i].as<P[i-1].ae-1e-6)bad('overlap '+k+' '+P[i-1].c.id+'/'+P[i].c.id+' '+P[i-1].ae+'>'+P[i].as);
    for(const c of t.clips||[]){const LL=c.envL&&c.envL[k]||[],F=c.env&&c.env[k]||[],own=P.filter(p=>p.c===c),cat=own.flatMap(p=>p.pts);
     if(LL.length){if(cat.length!==F.length||cat.some((q,i)=>q!==F[i]))bad('visible dots differ from pieces '+c.id+' '+k)}
     for(const L of LL){if(ids.has(L.id))bad('layer id twice '+L.id);ids.add(L.id);if(!L.pts.length)bad('empty layer');for(let i=1;i<L.pts.length;i++)if(L.pts[i].b<L.pts[i-1].b-1e-9)bad('layer dots out of order '+c.id);if(L.pts.some(q=>q.x))bad('edge dot stored in a layer')}
     for(const q of F){if(q.x)continue;const n=LL.filter(L=>L.pts.includes(q)).length;if(LL.length&&n!==1)bad('dot in '+n+' layers '+c.id+' '+k)}
     for(let i=1;i<F.length;i++)if(F[i].b<F[i-1].b-1e-9)bad('visible dots out of order '+c.id);
     /* what plays = what is drawn */
     const PL=tlPlay(c,k);for(let i=1;i<PL.length;i++)if(PL[i].b<PL[i-1].b-1e-9)bad('played dots out of order '+c.id+' '+k);
     for(let j=0;j<=16;j++){const b=c.len*(j+.37)/17,ab=c.start+b,p=P.find(g=>ab>g.as+2e-3&&ab<g.ae-2e-3&&!(g.c.envOff&&g.c.envOff[k]));if(!PL.length&&!p)continue;if(P.some(g=>Math.abs(ab-g.as)<4e-3||Math.abs(ab-g.ae)<4e-3))continue;
      const want=p?envAt(p.pts.map(q=>({...q,b:q.b+p.c.start-c.start})),b,ENVDEF[k]):ENVDEF[k],got=envAt(PL,b,ENVDEF[k]);if(Math.abs(want-got)>2e-3)bad('plays '+got.toFixed(3)+' but shows '+want.toFixed(3)+' at '+ab.toFixed(2)+' '+c.id+' '+k)}}}}};
 const go=(tag)=>{changed(false);chk(tag)};
 const vis=c=>JSON.stringify((c.env.vol||[]).filter(q=>!q.x).map(q=>[+q.b.toFixed(4),+q.v.toFixed(4)]));
 /* 1. the screenshot: one long envelope reaching over three clips, two shorter ones on the later clips */
 const c1=clip('c1',0,8,{vol:ramp(9,8,.2,.8)}),c2=clip('c2',10,8,{vol:ramp(5,8,.1,.6)}),c3=clip('c3',20,10,{vol:ramp(5,10,.9,.3)});A.clips=[c1,c2,c3];go('adopt');
 R.adopt=[c1,c2,c3].map(c=>c.envL.vol.length).join();
 {const L=c1.envL.vol[0];for(let i=1;i<=12;i++)L.pts.push({b:8+i*2,v:.5+.3*Math.sin(i)});L.s=0;L.e=32;tlDirty(c1,'vol');go('long under')}
 R.longUnder=tlLaneP(A,'vol').map(p=>p.c.id+':'+p.as+'-'+p.ae).join(' ');
 c1.envL.vol[0].z=tlTopZ();tlDirty(c1,'vol');go('long on top');R.longTop=tlLaneP(A,'vol').map(p=>p.c.id+':'+p.as+'-'+p.ae).join(' ');R.hiddenKept=c2.envL.vol[0].pts.length+','+c3.envL.vol[0].pts.length;
 c2.envL.vol[0].z=tlTopZ();tlDirty(c2,'vol');c3.envL.vol[0].z=tlTopZ();tlDirty(c3,'vol');go('short on top');const before=vis(c2);
 /* 2. edits of the visible dots by the old code: add, move, delete, replace the whole list */
 c2.env.vol.push({b:3.3,v:.77});go('add dot');R.added=c2.envL.vol[0].pts.some(q=>q.b===3.3);
 c2.env.vol.find(q=>q.b===3.3).v=.5;go('move dot');c2.env.vol.splice(c2.env.vol.findIndex(q=>q.b===3.3),1);go('delete dot');R.backAfterEdit=vis(c2)===before;
 {const n1=c1.envL.vol[0].pts.length;c1.env.vol=c1.env.vol.map(q=>({...q,v:q.v*.5}));go('replace list');R.hiddenAfterReplace=c1.envL.vol[0].pts.length===n1}
 c1.env.vol.push({b:13,v:.9});go('dot over neighbour');R.strayLayers=c1.envL.vol.length;
 /* 3. undo and redo */
 const snap=JSON.stringify(S.tracks.map(t=>t.clips.map(c=>[c.env,c.envL])));pushUndo();c2.envL.vol[0].pts.forEach(q=>q.v=1-q.v);delete c3.envL.vol;tlDirty(c2,'vol');tlDirty(c3,'vol');go('before undo');undo();chk('undo');
 R.undo=JSON.stringify(S.tracks.map(t=>t.clips.map(c=>[c.env,c.envL])))===snap;redo();chk('redo');undo();chk('undo2');
 /* 4. save and open again */
 {const file=JSON.stringify(S);restore(file);chk('reopen');R.reopen=JSON.stringify(S)===file}
 const T=()=>S.tracks[S.tracks.length-2],c=id=>all().find(x=>x[1].id===id)[1];
 /* 5. clip operations */
 {const t=T(),v0=[];for(let b=.5;b<32;b+=.73){const p=tlLaneP(t,'vol').find(g=>b>g.as+.01&&b<g.ae-.01);v0.push(p?envAt(p.pts,b-p.c.start,.5):null)}
  splitClip(t,c('c2'),14);go('split');const v1=[];for(let b=.5;b<32;b+=.73){const p=tlLaneP(t,'vol').find(g=>b>g.as+.01&&b<g.ae-.01);v1.push(p?envAt(p.pts,b-p.c.start,.5):null)}
  R.splitSame=v0.every((v,i)=>(v===null&&v1[i]===null)||(v!==null&&v1[i]!==null&&Math.abs(v-v1[i])<.02));R.clipsAfterSplit=t.clips.length}
 dupClip(T(),c('c3'));go('duplicate');{const k=JSON.parse(JSON.stringify(c('c1')));k.id='paste1';k.start=4;T().clips.push(k);go('paste over')}
 c('c3').start=6;go('clip moved over others');c('c3').start=40;go('clip moved away');c('c3').len=4;go('clip shortened');R.shortKeeps=c('c3').envL.vol[0].pts.length>=5;c('c3').len=10;go('clip lengthened');
 {const x=c('c3'),ad={env0:JSON.parse(JSON.stringify(x.env))};for(const sh of[1,2,3,1]){x.start=40+sh;x.len=10-sh;tlTrimL(x,ad,sh);chk('trim left '+sh)}x.start=40;x.len=10;tlTrimL(x,ad,0);go('trim back');R.trimKeeps=x.envL.vol[0].pts.length>=5}
 {const x=c('c3'),o=JSON.parse(JSON.stringify(x));x.len=o.len*1.5;x.env={};for(const k in o.env)x.env[k]=o.env[k].map(q=>({...q,b:q.b*1.5}));tlScale(x,o,1.5);go('stretch')}
 setBpm((S.bpm||120)+7);chk('tempo');
 /* 6. envelope moves with the pointer: drop one over another, then take it away again */
 V.x=-1;V.ppb=14;V.th=60;layoutRows();renderHeaders();dirty=true;await sl(300);
 {const t=T(),Bt=S.tracks[S.tracks.length-1];Bt.clips=[clip('cB',0,32,{vol:Array.from({length:16},(_,i)=>({b:1+i*2,v:.5+.2*Math.sin(i)}))})];go('track B');
  const RR=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:RR.left+x*z,clientY:RR.top+y*z}),o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},px=b=>X0+(b-V.x)*V.ppb,topOf=tt=>AY+TRY[S.tracks.indexOf(tt)]+V.th-V.y;
  const drag=async(ta,b0,tb,db,mods)=>{const gx=px(b0),gy=topOf(ta)+3,ty=topOf(tb)+3;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy),...mods}));for(let i=1;i<=6;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+db*V.ppb*i/6,gy+(ty-gy)*i/6),...mods}));await sl(25);chk('mid drag')}arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+db*V.ppb,ty),...mods}));await sl(80)};
  const grab=p=>{for(let b=p.as+.2;b<p.ae;b+=.1)if(!p.pts.some(q=>Math.abs(p.c.start+q.b-b)*V.ppb<8))return b;return p.as+.3};const cB=Bt.clips[0],orig=vis(cB),src=t.clips.find(x=>x.id==='c1'),srcB=tlLaneP(t,'vol').find(p=>p.c===src);
  if(srcB){const n0=(cB.envL.vol||[]).length;await drag(t,grab(srcB),Bt,8-srcB.as);chk('drop on B');R.dropLayers=cB.envL.vol.length-n0;R.dropPieces=tlLaneP(Bt,'vol').length;
   const top=tlLaneP(Bt,'vol').find(p=>p.L.z===Math.max(...cB.envL.vol.map(L=>L.z)));await drag(Bt,grab(top),t,60-top.as);chk('take away');R.restored=vis(cB)===orig;
   const p2=tlLaneP(Bt,'vol')[0];await drag(Bt,grab(p2),Bt,4,{altKey:true});chk('alt copy');R.copyLayers=cB.envL.vol.length;
   const p3=tlLaneP(Bt,'vol')[0];arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(px(grab(p3)),topOf(Bt)+3)}));arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(px(grab(p3)),topOf(Bt)+3)}));await sl(50);
   R.selected=TL.es.size;const nL=cB.envL.vol.length;document.dispatchEvent(new KeyboardEvent('keydown',{key:'Delete',bubbles:true}));await sl(50);chk('delete envelope');R.deleted=nL-(cB.envL&&cB.envL.vol||[]).length}
  /* resize a window with its tab: smaller hides dots, larger brings them back */
  {cB.envL={vol:[{id:'LX',z:tlTopZ(),pts:Array.from({length:16},(_,i)=>({b:1+i*2,v:.5+.2*Math.sin(i)}))}]};tlDirty(cB,'vol');go('reset B');const L=cB.envL.vol[0],full=vis(cB);
   TL.W={c:cB,k:'vol',t:Bt,lay:L,side:'e',s0:0,e0:32,p0:L.pts.map(q=>q.b),sn:tlSnap('vol'),x0:px(32)};tlEdgeMove(px(12),{shiftKey:true});chk('shrink');R.shrunk=cB.env.vol.filter(q=>!q.x).length;R.kept=L.pts.length;
   tlEdgeMove(px(32),{shiftKey:true});TL.W=null;go('grow back');R.grown=vis(cB)===full}}
 /* 7. random operations */
 let seed=7;const rnd=()=>(seed=(seed*1103515245+12345)&0x7fffffff)/0x7fffffff,pick=a=>a[Math.floor(rnd()*a.length)];let ops=0;
 for(let i=0;i<400;i++){const t=pick(S.tracks.filter(x=>(x.clips||[]).length)),cc=pick(t.clips),k=pick(['vol','pan']),op=Math.floor(rnd()*13),LL=cc.envL&&cc.envL[k];
  if(op===0){cc.env=cc.env||{};(cc.env[k]=cc.env[k]||[]).push({b:rnd()*cc.len,v:rnd()})}
  else if(op===1&&LL){const L=pick(LL),s=rnd()*24-8;L.s=s;L.e=s+1+rnd()*20;tlDirty(cc,k)}
  else if(op===2&&LL){pick(LL).z=tlTopZ();tlDirty(cc,k)}
  else if(op===3){cc.start=Math.max(0,cc.start+Math.round(rnd()*16-8));t.clips.forEach((x,j)=>{for(const y of t.clips)if(y!==x&&y.start<x.start+x.len&&y.start+y.len>x.start){/* clips may even overlap */}})}
  else if(op===4&&cc.len>2&&t.clips.length<14){splitClip(t,cc,cc.start+Math.max(.5,Math.min(cc.len-.5,Math.round(rnd()*cc.len))))}
  else if(op===5&&t.clips.length<14){dupClip(t,cc)}
  else if(op===6&&cc.env&&cc.env[k]&&cc.env[k].length){cc.env[k].splice(Math.floor(rnd()*cc.env[k].length),1)}
  else if(op===7&&cc.env&&cc.env[k]&&cc.env[k].length){const q=pick(cc.env[k]);q.v=rnd();if(rnd()<.3)q.b=Math.max(0,q.b+rnd()-.5)}
  else if(op===8&&cc.env&&cc.env[k]){cc.env[k]=cc.env[k].map(q=>({b:q.b,v:1-q.v}))}
  else if(op===9&&LL&&t.clips.length>1){const L=pick(LL),d=pick(t.clips.filter(x=>x!==cc)),i=LL.indexOf(L);LL.splice(i,1);if(!LL.length)delete cc.envL[k];tlDirty(cc,k);const W=L.s==null?{s:0,e:cc.len}:L,sh=cc.start-d.start+Math.round(rnd()*8-4);const n={id:L.id,z:tlTopZ(),pts:L.pts.map(q=>({...q,b:q.b+sh})),s:W.s+sh,e:W.e+sh};((d.envL=d.envL||{})[k]=d.envL[k]||[]).push(n);tlDirty(d,k)}
  else if(op===10){pushUndo();if(LL){delete cc.envL[k];tlDirty(cc,k)}changed(false);chk('pre-undo '+i);undo()}
  else if(op===11){cc.len=Math.max(1,cc.len+Math.round(rnd()*6-3))}
  else if(op===12){restore(JSON.stringify(S))}
  else continue;ops++;go('random '+i+' op '+op)}
 R.ops=ops;R.layers=all().reduce((n,[t,x])=>n+Object.values(x.envL||{}).reduce((m,l)=>m+l.length,0),0);
 /* 8. cost of the normalise step on this song */
 {const t0=performance.now();for(let i=0;i<200;i++)tlNormAll();R.normMs=+((performance.now()-t0)/200).toFixed(3)}
 /* 9. playing: the clip chain asks the lane what to play */
 try{pos=0;toggle();await sl(700);toggle();R.played=true}catch(e){R.played=String(e).slice(0,200)}
 R.fail=fail.slice(0,12);R.nfail=fail.length;return JSON.stringify(R)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:errs.append(m.text[:300]) if m.type=='error' and 'task TLA' in m.text else None)
  pg.goto('http://localhost:8798/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",JS));b.close()
srv.kill()
for k,v in r.items():print(k,v)
print('errors',errs[:6])
ok=r['nfail']==0 and not errs and r['undo'] and r['reopen'] and r['splitSame'] and r['backAfterEdit'] and r['hiddenAfterReplace'] and r.get('restored') and r.get('grown') and r['shortKeeps'] and r['trimKeeps']
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
